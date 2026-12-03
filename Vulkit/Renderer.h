#pragma once
#include "VulkanCommon.h"
#include <cstdint>
#include <functional>
#include <vector>

class Device;
class RenderPass;
struct RenderPassInfo;
class SwapChain;

class Renderer {
public:
    static constexpr std::uint32_t framesInFlight = 2;

    struct Frame {
        vk::Extent2D extent;
        std::uint32_t frameIndex;

        [[nodiscard]] RenderPass beginRenderPass(const RenderPassInfo& info) const;

    private:
        friend class Renderer;

        Frame(const vk::raii::CommandBuffer& commandBuffer, vk::ImageView swapChainImageView,
            vk::Extent2D extent, std::uint32_t frameIndex);

        const vk::raii::CommandBuffer& commandBuffer;
        vk::ImageView swapChainImageView;
    };

    enum class FrameResult {
        Presented,
        RecreateSwapChain
    };

    explicit Renderer(const Device& device);
    FrameResult drawFrame(const SwapChain& swapChain, const std::function<void(const Frame&)>& record);

private:
    struct FrameSync {
        vk::raii::Semaphore imageAvailable;
        vk::raii::Fence inFlight;
    };

    const Device& device;
    vk::raii::CommandPool commandPool = nullptr;
    std::vector<vk::raii::CommandBuffer> commandBuffers;
    std::vector<FrameSync> frames;
    std::uint32_t frameIndex = 0;
};
