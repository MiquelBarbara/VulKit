#include "Renderer.h"
#include "RenderPass.h"
#include "SwapChain.h"
#include "VulkanDevice.h"
#include <limits>
#include <stdexcept>

Renderer::Frame::Frame(const vk::raii::CommandBuffer& commandBuffer, vk::ImageView swapChainImageView,
    vk::Extent2D extent, std::uint32_t frameIndex)
    : extent(extent), frameIndex(frameIndex), commandBuffer(commandBuffer), swapChainImageView(swapChainImageView)
{
}

RenderPass Renderer::Frame::beginRenderPass(const RenderPassInfo& info) const
{
    return RenderPass(commandBuffer, swapChainImageView, extent, frameIndex, info);
}

Renderer::Renderer(const Device& device) : device(device)
{
    const vk::CommandPoolCreateInfo poolInfo{
        .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = device.QueueFamilyIndex()
    };
    commandPool = vk::raii::CommandPool(device.Logic(), poolInfo);

    const vk::CommandBufferAllocateInfo allocation{
        .commandPool = *commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = framesInFlight
    };
    commandBuffers = vk::raii::CommandBuffers(device.Logic(), allocation);

    frames.reserve(framesInFlight);
    for (std::uint32_t i = 0; i < framesInFlight; ++i)
    {
        frames.push_back({
            vk::raii::Semaphore(device.Logic(), vk::SemaphoreCreateInfo{}),
            vk::raii::Fence(device.Logic(), vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled})
        });
    }
}

Renderer::FrameResult Renderer::drawFrame(const SwapChain& swapChain, const std::function<void(const Frame&)>& record)
{
    constexpr auto timeout = std::numeric_limits<std::uint64_t>::max();
    const auto& sync = frames[frameIndex];
    if (device.Logic().waitForFences(*sync.inFlight, vk::True, timeout) != vk::Result::eSuccess)
    {
        throw std::runtime_error("failed to wait for frame fence");
    }

    const auto& chain = swapChain.getSwapChain();
    const auto [acquireResult, imageIndex] = chain.acquireNextImage(timeout, *sync.imageAvailable, nullptr);
    if (acquireResult == vk::Result::eErrorOutOfDateKHR)
    {
        return FrameResult::RecreateSwapChain;
    }
    if (acquireResult != vk::Result::eSuccess && acquireResult != vk::Result::eSuboptimalKHR)
    {
        throw std::runtime_error("failed to acquire swapchain image");
    }

    const auto& texture = swapChain.getTextures()[imageIndex];
    const auto& commandBuffer = commandBuffers[frameIndex];
    commandBuffer.reset();
    commandBuffer.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

    vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        .dstStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        .dstAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
        .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
        .image = texture.GetImage(),
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}
    };
    const vk::DependencyInfo dependency{.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier};
    commandBuffer.pipelineBarrier2(dependency);

    record({commandBuffer, texture.GetImageView(), swapChain.getSwapChainExtent(), frameIndex});

    barrier.srcAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite;
    barrier.dstStageMask = vk::PipelineStageFlagBits2::eBottomOfPipe;
    barrier.dstAccessMask = {};
    barrier.oldLayout = vk::ImageLayout::eColorAttachmentOptimal;
    barrier.newLayout = vk::ImageLayout::ePresentSrcKHR;
    commandBuffer.pipelineBarrier2(dependency);
    commandBuffer.end();

    const auto& renderFinished = swapChain.getRenderFinishedSemaphore(imageIndex);
    const vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
    const vk::SubmitInfo submission{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*sync.imageAvailable,
        .pWaitDstStageMask = &waitStage,
        .commandBufferCount = 1,
        .pCommandBuffers = &*commandBuffer,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &*renderFinished
    };
    device.Logic().resetFences(*sync.inFlight);
    device.Queue().submit(submission, *sync.inFlight);
    frameIndex = (frameIndex + 1) % framesInFlight;

    const vk::PresentInfoKHR presentation{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*renderFinished,
        .swapchainCount = 1,
        .pSwapchains = &*chain,
        .pImageIndices = &imageIndex
    };
    const auto presentResult = device.Queue().presentKHR(presentation);
    if (presentResult == vk::Result::eErrorOutOfDateKHR || presentResult == vk::Result::eSuboptimalKHR ||
        acquireResult == vk::Result::eSuboptimalKHR)
    {
        return FrameResult::RecreateSwapChain;
    }
    return FrameResult::Presented;
}
