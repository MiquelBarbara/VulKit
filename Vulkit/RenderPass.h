#pragma once
#include "Renderer.h"

class DescriptorSets;
class GraphicsPipeline;
class Mesh;
struct RenderTarget;

struct RenderPassInfo {
    const RenderTarget& target;
    vk::ClearColorValue clearColor{0.0f, 0.0f, 0.0f, 1.0f};
    vk::ClearDepthStencilValue clearDepth{1.0f, 0};
};

class RenderPass {
public:
    ~RenderPass();

    RenderPass(const RenderPass&) = delete;
    RenderPass& operator=(const RenderPass&) = delete;

    void bindPipeline(const GraphicsPipeline& pipeline) const;
    void bindResources(const DescriptorSets& resources) const;
    void drawIndexed(const Mesh& mesh) const;

private:
    friend struct Renderer::Frame;

    RenderPass(const vk::raii::CommandBuffer& commandBuffer, vk::ImageView swapChainImageView,
        vk::Extent2D extent, std::uint32_t frameIndex, const RenderPassInfo& info);

    const vk::raii::CommandBuffer& commandBuffer;
    std::uint32_t frameIndex;
};
