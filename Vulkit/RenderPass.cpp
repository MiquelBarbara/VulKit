#include "RenderPass.h"
#include "DescriptorSets.h"
#include "GraphicsPipeline.h"
#include "Mesh.h"
#include "Texture.h"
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

RenderPass::RenderPass(const vk::raii::CommandBuffer& commandBuffer, vk::Extent2D extent,
    std::uint32_t frameIndex, const RenderPassInfo& info)
    : commandBuffer(commandBuffer), frameIndex(frameIndex)
{
    constexpr auto depthStages = vk::PipelineStageFlagBits2::eEarlyFragmentTests
        | vk::PipelineStageFlagBits2::eLateFragmentTests;
    constexpr auto depthWrite = vk::AccessFlagBits2::eDepthStencilAttachmentWrite;
    constexpr auto colorWrite = vk::AccessFlagBits2::eColorAttachmentWrite;
    const std::array barriers{
        attachmentBarrier(info.depth, vk::ImageAspectFlagBits::eDepth, vk::ImageLayout::eDepthAttachmentOptimal,
            depthStages, depthWrite, vk::AccessFlagBits2::eDepthStencilAttachmentRead | depthWrite),
        attachmentBarrier(info.color, vk::ImageAspectFlagBits::eColor, vk::ImageLayout::eColorAttachmentOptimal,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput, colorWrite, colorWrite)
    };
    const vk::DependencyInfo dependency{
        .imageMemoryBarrierCount = static_cast<std::uint32_t>(barriers.size()),
        .pImageMemoryBarriers = barriers.data()
    };
    commandBuffer.pipelineBarrier2(dependency);

    const vk::RenderingAttachmentInfo color{
        .imageView = info.color.GetImageView(),
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .resolveMode = info.resolveImageView ? vk::ResolveModeFlagBits::eAverage : vk::ResolveModeFlagBits::eNone,
        .resolveImageView = info.resolveImageView,
        .resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = info.clearColor
    };
    const vk::RenderingAttachmentInfo depth{
        .imageView = info.depth.GetImageView(),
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
