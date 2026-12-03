#include "DescriptorSets.h"
#include "GraphicsPipeline.h"
#include "Renderer.h"
#include "RenderPass.h"
#include "Shader.h"
#include "VulkanDevice.h"
#include "SwapChain.h"
#include "Window.h"
#include <memory>
#include <iostream>
#include <fstream>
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
constexpr uint32_t transformBinding = 0;
constexpr uint32_t textureBinding = 1;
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

static std::vector<uint32_t> readSpirv(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("failed to open shader: " + filename);
    }

    const auto byteCount = static_cast<std::streamoff>(file.tellg());
    constexpr auto wordSize = static_cast<std::streamoff>(sizeof(uint32_t));
    if (byteCount <= 0 || byteCount % wordSize != 0) {
        throw std::runtime_error("invalid SPIR-V file size: " + filename);
    }

    std::vector<uint32_t> code(static_cast<size_t>(byteCount / wordSize));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(code.data()), static_cast<std::streamsize>(byteCount))) {
        throw std::runtime_error("failed to read shader: " + filename);
    }
    return code;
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

    void createGraphicsPipeline()
    {
        const auto shader = gpu.createShader(readSpirv("shaders/slang.spv"));
        const std::array vertexBindings{Vertex::getBindingDescription()};
        const auto vertexAttributes = Vertex::getAttributeDescriptions();
        const std::array descriptorBindings{
            vk::DescriptorSetLayoutBinding{
                .binding = transformBinding,
                .descriptorType = vk::DescriptorType::eUniformBuffer,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eVertex
            },
            vk::DescriptorSetLayoutBinding{
                .binding = textureBinding,
                .descriptorType = vk::DescriptorType::eCombinedImageSampler,
                .descriptorCount = 1,
                .stageFlags = vk::ShaderStageFlagBits::eFragment
            }
        };

        graphicsPipeline.emplace(gpu.createGraphicsPipeline({
            .vertexShader = shader,
            .fragmentShader = shader,
            .vertexEntryPoint = "vertMain",
            .fragmentEntryPoint = "fragMain",
            .vertexBindings = vertexBindings,
            .vertexAttributes = vertexAttributes,
            .descriptorBindings = descriptorBindings,
            .colorFormat = swapChain->getSwapChainSurfaceFormat().format,
            .depthFormat = depthFormat,
            .samples = msaaSamples
        }));
    }

    void recordScene(const Renderer::Frame& frame)
    {
        auto pass = frame.beginRenderPass({
            .color = *colorTexture,
            .depth = *depthTexture,
            .resolveImageView = frame.swapChainImageView
        });
        pass.bindPipeline(*graphicsPipeline);
        pass.bindResources(*descriptorSets);
        pass.drawIndexed(*mesh);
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

    void createDescriptorSets()
    {
        descriptorSets.emplace(gpu.createDescriptorSets(*graphicsPipeline, Renderer::framesInFlight));
        for (uint32_t frame = 0; frame < Renderer::framesInFlight; ++frame)
        {
            descriptorSets->setUniformBuffer(frame, transformBinding, uniformBuffers[frame], sizeof(UniformBufferObject));
            descriptorSets->setTextureSampler(frame, textureBinding, *texture);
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
        depthFormat = findDepthFormat();
        createGraphicsPipeline();
        createColorResources();
        createDepthResources();
        loadTexture();
        loadModel();
        createUniformBuffers();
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
        const vk::Format previousColorFormat = swapChain->getSwapChainSurfaceFormat().format;
        createSwapChainResources();
        if (swapChain->getSwapChainSurfaceFormat().format != previousColorFormat)
        {
            descriptorSets.reset();
            createGraphicsPipeline();
            createDescriptorSets();
        }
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

    std::optional<GraphicsPipeline> graphicsPipeline;

    std::optional<Mesh> mesh;
    std::optional<Texture> texture;

    std::vector<Buffer> uniformBuffers;
    std::vector<void*> uniformBuffersMapped;

    std::optional<DescriptorSets> descriptorSets;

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
