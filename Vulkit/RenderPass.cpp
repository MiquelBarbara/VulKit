#include "RenderPass.h"
#include "DescriptorSets.h"
#include "GraphicsPipeline.h"
#include "Mesh.h"
#include "RenderTarget.h"
#include <array>

namespace {
vk::ImageMemoryBarrier2 attachmentBarrier(const Texture& texture, vk::ImageAspectFlagBits aspect,
    vk::ImageLayout layout, vk::PipelineStageFlags2 stages, vk::AccessFlags2 previousAccess,
    vk::AccessFlags2 nextAccess)
{
    return {
        .srcStageMask = stages,
        .srcAccessMask = previousAccess,
        .dstStageMask = stages,
        .dstAccessMask = nextAccess,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = layout,
        .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
        .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
        .image = texture.GetImage(),
        .subresourceRange = {.aspectMask = aspect, .levelCount = 1, .layerCount = 1}
    };
}
}

RenderPass::RenderPass(const vk::raii::CommandBuffer& commandBuffer, vk::ImageView swapChainImageView,
    vk::Extent2D extent, std::uint32_t frameIndex, const RenderPassInfo& info)
    : commandBuffer(commandBuffer), frameIndex(frameIndex)
{
    constexpr auto depthStages = vk::PipelineStageFlagBits2::eEarlyFragmentTests
        | vk::PipelineStageFlagBits2::eLateFragmentTests;
    constexpr auto depthWrite = vk::AccessFlagBits2::eDepthStencilAttachmentWrite;
    std::array<vk::ImageMemoryBarrier2, 2> barriers{
        attachmentBarrier(info.target.depth, vk::ImageAspectFlagBits::eDepth, vk::ImageLayout::eDepthAttachmentOptimal,
            depthStages, depthWrite, vk::AccessFlagBits2::eDepthStencilAttachmentRead | depthWrite)
    };
    std::uint32_t barrierCount = 1;

    vk::RenderingAttachmentInfo color{
        .imageView = swapChainImageView,
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = info.clearColor
    };
    if (const auto& multisampledColor = info.target.multisampledColor)
    {
        constexpr auto colorWrite = vk::AccessFlagBits2::eColorAttachmentWrite;
        barriers[barrierCount++] = attachmentBarrier(*multisampledColor, vk::ImageAspectFlagBits::eColor,
            vk::ImageLayout::eColorAttachmentOptimal, vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            colorWrite, colorWrite);
        color.imageView = multisampledColor->GetImageView();
        color.resolveMode = vk::ResolveModeFlagBits::eAverage;
        color.resolveImageView = swapChainImageView;
        color.resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal;
    }
    const vk::DependencyInfo dependency{
        .imageMemoryBarrierCount = barrierCount,
        .pImageMemoryBarriers = barriers.data()
    };
    commandBuffer.pipelineBarrier2(dependency);

    const vk::RenderingAttachmentInfo depth{
        .imageView = info.target.depth.GetImageView(),
        .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eDontCare,
        .clearValue = info.clearDepth
    };
    const vk::RenderingInfo rendering{
        .renderArea = {.offset = {0, 0}, .extent = extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
        .pDepthAttachment = &depth
    };
    commandBuffer.beginRendering(rendering);

    const auto width = static_cast<float>(extent.width);
    const auto height = static_cast<float>(extent.height);
    commandBuffer.setViewport(0, vk::Viewport(0.0f, height, width, -height, 0.0f, 1.0f));
    commandBuffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), extent));
}

RenderPass::~RenderPass()
{
    commandBuffer.endRendering();
}

void RenderPass::bindPipeline(const GraphicsPipeline& pipeline) const
{
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline.getPipeline());
}

void RenderPass::bindResources(const DescriptorSets& resources) const
{
    resources.bind(commandBuffer, frameIndex);
}

void RenderPass::drawIndexed(const Mesh& mesh) const
{
    commandBuffer.bindVertexBuffers(0, mesh.getVertexBuffer(), {0});
    commandBuffer.bindIndexBuffer(mesh.getIndexBuffer(), 0, mesh.getIndexType());
    commandBuffer.drawIndexed(mesh.getIndexCount(), 1, 0, 0, 0);
}
